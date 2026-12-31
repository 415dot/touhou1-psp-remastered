#include "data_file.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <malloc.h>

#ifdef __psp__
#include <pspkernel.h>
#endif

namespace {

constexpr uint32_t VERSION = 2;
constexpr uint32_t ALIGNMENT = 64;
constexpr uint32_t ENTRIES_MAX = 1024;

struct Header {
	char magic[8];
	uint32_t version;
	uint32_t count;
};

struct Entry {
	char name[16];
	uint32_t offset;
	uint32_t size;
	uint32_t group;
};

// Group 0 stays in memory. Every other group (title, one scene, or one ending)
// shares a single buffer sized to the largest non-resident group so a PSP-1000
// never holds more than resident + one group at a time.
uint8_t *data = nullptr;
uint32_t data_size = 0;
char file_path[256];

struct Range {
	uint32_t start = UINT32_MAX;
	uint32_t end = 0;

	bool empty() const { return (end <= start); }
	uint32_t size() const { return (empty() ? 0 : (end - start)); }
	bool contains(const Entry &e) const {
		return ((e.offset >= start) && ((e.offset + e.size) <= end));
	}
};

uint8_t *group_buf = nullptr;
uint32_t group_capacity = 0;
Range group_loaded;
uint32_t group_id = 0;

const Header &header() {
	return *reinterpret_cast<const Header *>(data);
}

const Entry *entries() {
	return reinterpret_cast<const Entry *>(data + sizeof(Header));
}

Range range_of(const Entry *entries, uint32_t count, uint32_t group) {
	Range range;
	for (uint32_t i = 0; i < count; i++) {
		const Entry &e = entries[i];
		if (e.group == group) {
			range.start = ((e.offset < range.start) ? e.offset : range.start);
			const uint32_t end = (e.offset + e.size);
			range.end = ((end > range.end) ? end : range.end);
		}
	}
	return range;
}

bool valid_header(const Header &h, uint32_t file_size) {
	return (
		!std::memcmp(h.magic, "TH01PACK", 8) && (h.version == VERSION) &&
		(h.count <= ENTRIES_MAX) &&
		(h.count <= ((file_size - sizeof(Header)) / sizeof(Entry)))
	);
}

// Finds out how much of the file stays in memory and checks that resident entries
// come before non-resident groups and each non-resident group is contiguous.
uint32_t base_size_of(const Entry *entries, uint32_t count, uint32_t file_size) {
	uint32_t base = file_size;
	const uint32_t table_end = (sizeof(Header) + (count * sizeof(Entry)));
	for (uint32_t i = 0; i < count; i++) {
		const Entry &e = entries[i];
		if (
			(e.offset % ALIGNMENT) || (e.offset < table_end) ||
			(e.offset > file_size) || (e.size > (file_size - e.offset))
		) {
			return 0;
		}
		if ((e.group != 0) && (e.offset < base)) {
			base = e.offset;
		}
	}
	for (uint32_t i = 0; i < count; i++) {
		const Entry &e = entries[i];
		if ((e.group == 0) && ((e.offset + e.size) > base)) {
			return 0;
		}
	}
	// Each non-resident group must occupy one range that no other entry enters.
	for (uint32_t i = 0; i < count; i++) {
		const uint32_t g = entries[i].group;
		if (g == 0) {
			continue;
		}
		const Range range = range_of(entries, count, g);
		for (uint32_t j = 0; j < count; j++) {
			const Entry &other = entries[j];
			if (other.group == g) {
				continue;
			}
			const uint32_t other_end = (other.offset + other.size);
			if ((other.offset < range.end) && (other_end > range.start)) {
				return 0;
			}
		}
	}
	return ((base < table_end) ? 0 : base);
}

const uint8_t *bytes(const Entry &e) {
	if (e.group == 0) {
		return (data + e.offset);
	}
	return (
		((e.group == group_id) && group_loaded.contains(e))
			? (group_buf + (e.offset - group_loaded.start))
			: nullptr
	);
}

void unload() {
	std::free(data);
	std::free(group_buf);
	data = group_buf = nullptr;
	data_size = group_capacity = 0;
	group_loaded = {};
	group_id = 0;
}

bool read_table(FILE *file, uint32_t file_size) {
	Header h;
	if ((file_size < sizeof(h)) || (std::fread(&h, sizeof(h), 1, file) != 1)) {
		return false;
	}
	if (!valid_header(h, file_size)) {
		return false;
	}
	auto *table = static_cast<Entry *>(std::malloc((h.count + 1) * sizeof(Entry)));
	if (table && (std::fread(table, sizeof(Entry), h.count, file) == h.count)) {
		data_size = base_size_of(table, h.count, file_size);
		if (data_size > 0) {
			for (uint32_t i = 0; i < h.count; i++) {
				if (table[i].group != 0) {
					const uint32_t size = range_of(table, h.count, table[i].group).size();
					group_capacity = ((size > group_capacity) ? size : group_capacity);
				}
			}
		}
	}
	std::free(table);
	return (data_size > 0);
}

const Entry *find(const char *name) {
	if (data) {
		for (uint32_t i = 0; i < header().count; i++) {
			const Entry &e = entries()[i];
			if (
				((e.group == 0) || (e.group == group_id)) &&
				!std::strncmp(e.name, name, sizeof(Entry::name))
			) {
				return &e;
			}
		}
	}
	return nullptr;
}

template <class T> const T *find_exact(const char *name) {
	const Entry *e = find(name);
	return ((e && (e->size == sizeof(T)))
		? reinterpret_cast<const T *>(bytes(*e))
		: nullptr
	);
}

}

data_file::Status data_file::load(const char *path) {
	unload();
	FILE *file = std::fopen(path, "rb");
	if (!file) {
		return Status::MISSING;
	}
	std::snprintf(file_path, sizeof(file_path), "%s", path);
	std::fseek(file, 0, SEEK_END);
	const long size = std::ftell(file);
	std::fseek(file, 0, SEEK_SET);
	bool complete = ((size > 0) && read_table(file, size));
	if (complete) {
		data = static_cast<uint8_t *>(memalign(ALIGNMENT, data_size));
		std::fseek(file, 0, SEEK_SET);
		complete = (data && (std::fread(data, 1, data_size, file) == data_size));
	}
	std::fclose(file);
	if (complete && group_capacity) {
		// Taken at once, before the memory is split up into small pieces.
		group_buf = static_cast<uint8_t *>(memalign(ALIGNMENT, group_capacity));
		complete = (group_buf != nullptr);
	}
	if (!complete) {
		unload();
		return Status::DAMAGED;
	}
#ifdef __psp__
	// The graphics chip reads memory directly, behind the CPU's cache.
	sceKernelDcacheWritebackRange(data, data_size);
#endif
	return Status::OK;
}

bool data_file::load_group(Group group) {
	const uint32_t id = static_cast<uint32_t>(group);
	if (!data || (id == 0)) {
		return (data != nullptr);
	}
	const Range wanted = range_of(entries(), header().count, id);
	if (wanted.empty() || !group_buf) {
		return false;
	}
	if ((group_id == id) && (wanted.start == group_loaded.start) && (wanted.end == group_loaded.end)) {
		return true;
	}
	group_loaded = {};
	group_id = 0;
	FILE *file = std::fopen(file_path, "rb");
	if (!file) {
		return false;
	}
	const bool complete = (
		(std::fseek(file, wanted.start, SEEK_SET) == 0) &&
		(std::fread(group_buf, 1, wanted.size(), file) == wanted.size())
	);
	std::fclose(file);
	if (complete) {
		group_loaded = wanted;
		group_id = id;
#ifdef __psp__
		sceKernelDcacheWritebackRange(group_buf, wanted.size());
#endif
	}
	return complete;
}

uint32_t data_file::resident_size() {
	return data_size;
}

uint32_t data_file::peak_size() {
	return (data_size + group_capacity);
}

const data_file::Picture *data_file::picture(const char *name) {
	return find_exact<Picture>(name);
}

const data_file::Sheet *data_file::sheet(const char *name) {
	const Entry *e = find(name);
	if (!e || (e->size < sizeof(Sheet))) {
		return nullptr;
	}
	const auto *found = bytes(*e);
	if (!found) {
		return nullptr;
	}
	const auto *sheet = reinterpret_cast<const Sheet *>(found);
	if (
		!sheet->cell_w || !sheet->cell_h || !sheet->count ||
		(sheet->columns != (SHEET_W / sheet->cell_w))
	) {
		return nullptr;
	}
	const uint32_t rows = (
		(sheet->count + sheet->columns - 1) / sheet->columns
	);
	const uint32_t bytes = (rows * sheet->cell_h * (SHEET_W / 2));
	return ((e->size == (sizeof(Sheet) + bytes)) ? sheet : nullptr);
}

const clip::Clip *data_file::clip(const char *name) {
	const Entry *e = find(name);
	if (!e || (e->size < sizeof(clip::Clip))) {
		return nullptr;
	}
	const auto *found = bytes(*e);
	if (!found) {
		return nullptr;
	}
	return (clip::valid(*reinterpret_cast<const clip::Clip *>(found), e->size)
		? reinterpret_cast<const clip::Clip *>(found)
		: nullptr
	);
}

const SceneData *data_file::scene(int number) {
	char name[16];
	std::snprintf(name, sizeof(name), "scene%d.stages", number);
	return find_exact<SceneData>(name);
}

const EndingText *data_file::ending_text() {
	return find_exact<EndingText>("end.text");
}
