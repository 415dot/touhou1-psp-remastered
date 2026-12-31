// Checks that damaged data files are refused instead of crashing the program.
#include <cstdio>
#include <cstring>
#include <vector>

#include "../src/data_file.hpp"

using data_file::Group;
using data_file::Status;

static int failures = 0;

static void check(bool ok, const char *what) {
	if (!ok) {
		std::printf("FAILED: %s\n", what);
		failures++;
	}
}

static Status load_bytes(const std::vector<uint8_t> &bytes) {
	const char *path = "build/data_file_test.dat";
	FILE *file = std::fopen(path, "wb");
	if (!bytes.empty()) {
		std::fwrite(bytes.data(), 1, bytes.size(), file);
	}
	std::fclose(file);
	return data_file::load(path);
}

static void put_entry(
	std::vector<uint8_t> &buf, int index, const char *name,
	uint32_t offset, uint32_t size, uint32_t group
) {
	uint8_t *at = &buf[16 + (28 * index)];
	std::strncpy(reinterpret_cast<char *>(at), name, 15);
	const uint32_t fields[] = { offset, size, group };
	std::memcpy(at + 16, fields, sizeof(fields));
}

int main(int argc, char **argv) {
	const uint32_t size = sizeof(data_file::Picture);
	std::vector<uint8_t> good(64 + size);
	const uint32_t header[] = { 2, 1 };
	std::memcpy(&good[0], "TH01PACK", 8);
	std::memcpy(&good[8], header, 8);
	put_entry(good, 0, "title", 64, size, 0);

	check(data_file::load("build/no_such_file") == Status::MISSING, "missing");
	check(load_bytes(good) == Status::OK, "good file");
	check(data_file::picture("title") != nullptr, "picture is found");
	check(data_file::picture("other") == nullptr, "unknown name");

	check(data_file::sheet("title") == nullptr, "picture is not a sheet");
	check(data_file::clip("title") == nullptr, "picture is not a sound");
	check(data_file::scene(0) == nullptr, "scene is missing");

	auto bad = good;
	bad.pop_back();
	check(load_bytes(bad) == Status::DAMAGED, "cut short");
	check(data_file::picture("title") == nullptr, "nothing left after damage");
	bad = good;
	bad[0] = 'X';
	check(load_bytes(bad) == Status::DAMAGED, "wrong magic");
	bad = good;
	bad[8] = 1;
	check(load_bytes(bad) == Status::DAMAGED, "wrong version");
	bad = good;
	bad[15] = 0xFF;
	check(load_bytes(bad) == Status::DAMAGED, "too many entries");
	bad = good;
	bad[35] = 0xFF;
	check(load_bytes(bad) == Status::DAMAGED, "offset outside the file");
	check(load_bytes({}) == Status::DAMAGED, "empty file");

	// Non-resident groups share one buffer; loading one forgets the previous.
	const uint32_t pic = sizeof(data_file::Picture);
	const uint32_t pic_pad = ((pic + 63) / 64) * 64;
	const uint32_t g_title = 128;
	const uint32_t g_scene = g_title + pic_pad;
	std::vector<uint8_t> grouped(g_scene + pic_pad);
	const uint32_t header_g[] = { 2, 2 };
	std::memcpy(&grouped[0], "TH01PACK", 8);
	std::memcpy(&grouped[8], header_g, 8);
	put_entry(grouped, 0, "title", g_title, pic, static_cast<uint32_t>(Group::TITLE));
	put_entry(grouped, 1, "scene0", g_scene, pic, static_cast<uint32_t>(data_file::scene_group(0)));
	check(load_bytes(grouped) == Status::OK, "grouped file");
	check(data_file::picture("title") == nullptr, "unloaded group returns null");
	check(data_file::load_group(Group::TITLE), "load title group");
	check(data_file::picture("title") != nullptr, "title group entry found");
	check(data_file::picture("scene0") == nullptr, "other group still null");
	check(data_file::load_group(data_file::scene_group(0)), "load scene 0 group");
	check(data_file::picture("scene0") != nullptr, "scene 0 group entry found");
	check(data_file::picture("title") == nullptr, "previous group forgotten");
	check(!data_file::load_group(data_file::scene_group(1)), "missing group fails");

	// Two non-resident groups sharing an entry name resolve to whichever group is loaded.
	const uint32_t g_end1 = 128;
	const uint32_t g_end2 = (g_end1 + pic_pad);
	std::vector<uint8_t> shared(g_end2 + pic_pad);
	const uint32_t header_s[] = { 2, 2 };
	std::memcpy(&shared[0], "TH01PACK", 8);
	std::memcpy(&shared[8], header_s, 8);
	put_entry(shared, 0, "ed1a", g_end1, pic, static_cast<uint32_t>(Group::ENDING_JIGOKU));
	put_entry(shared, 1, "ed1a", g_end2, pic, static_cast<uint32_t>(Group::ENDING_MAKAI));
	shared[g_end1] = 11;
	shared[g_end2] = 22;
	check(load_bytes(shared) == Status::OK, "shared-name file");
	check(data_file::picture("ed1a") == nullptr, "shared name null before load");
	check(data_file::load_group(Group::ENDING_JIGOKU), "load first shared group");
	const auto *p1 = data_file::picture("ed1a");
	check(p1 && (p1->width == 11), "shared name resolves to first group");
	check(data_file::load_group(Group::ENDING_MAKAI), "load second shared group");
	const auto *p2 = data_file::picture("ed1a");
	check(p2 && (p2->width == 22), "shared name resolves to second group");

	// Resident entry after a group is rejected.
	std::vector<uint8_t> bad_order(64 * 5);
	const uint32_t header_2[] = { 2, 2 };
	std::memcpy(&bad_order[0], "TH01PACK", 8);
	std::memcpy(&bad_order[8], header_2, 8);
	put_entry(bad_order, 0, "song0.stage", 128, 64, 10);
	put_entry(bad_order, 1, "title", 192, 64, 0);
	check(load_bytes(bad_order) == Status::DAMAGED, "resident entry after group");

	// Interleaved non-resident groups are rejected.
	std::vector<uint8_t> interleaved(64 * 6);
	const uint32_t header_3[] = { 2, 3 };
	std::memcpy(&interleaved[0], "TH01PACK", 8);
	std::memcpy(&interleaved[8], header_3, 8);
	put_entry(interleaved, 0, "a", 128, 64, 1);
	put_entry(interleaved, 1, "b", 192, 64, 10);
	put_entry(interleaved, 2, "c", 256, 64, 1);
	check(load_bytes(interleaved) == Status::DAMAGED, "interleaved groups");

	if (argc > 1) {
		check(data_file::load(argv[1]) == Status::OK, "real TH01.DAT loads");
		const uint32_t res = data_file::resident_size();
		const uint32_t peak = data_file::peak_size();
		std::printf(
			"TH01.DAT resident=%u bytes (%.2f MB), peak=%u bytes (%.2f MB)\n",
			res, res / (1024.0 * 1024.0), peak, peak / (1024.0 * 1024.0)
		);
		check(peak <= (17u * 1024 * 1024), "peak size <= 17 MB");
		check(data_file::load_group(Group::TITLE), "real title group");
		check(data_file::clip("song.title") != nullptr, "real song.title");
		check(data_file::sheet("missiles") != nullptr, "real missiles sheet");
		check(data_file::load_group(data_file::scene_group(0)), "real scene 0 group");
		check(data_file::picture("scene0") != nullptr, "real scene0 picture");
		check(data_file::picture("scene0.boss") != nullptr, "real scene0.boss picture");
		check(data_file::sheet("singyoku") != nullptr, "real singyoku sheet");
		check(data_file::scene(0) != nullptr, "real scene0 stages");
		check(data_file::clip("song0.stage") != nullptr, "real song0.stage");
		check(data_file::clip("song0.boss") != nullptr, "real song0.boss");
		check(data_file::load_group(data_file::scene_group(1)), "real scene 1 group");
		check(data_file::picture("scene1") != nullptr, "real scene1 picture");
		check(data_file::picture("scene1.boss") != nullptr, "real scene1.boss picture");
		check(data_file::sheet("yuugenmagan") != nullptr, "real yuugenmagan sheet");
		check(data_file::scene(1) != nullptr, "real scene1 stages");
		check(data_file::clip("song1.stage") != nullptr, "real song1.stage");
		check(data_file::clip("song1.boss") != nullptr, "real song1.boss");
		check(data_file::load_group(data_file::scene_group(2)), "real scene 2 group");
		check(data_file::picture("scene2") != nullptr, "real scene2 picture");
		check(data_file::picture("scene2.boss") != nullptr, "real scene2.boss picture");
		check(data_file::sheet("mima") != nullptr, "real mima sheet");
		check(data_file::sheet("mima.anim") != nullptr, "real mima.anim sheet");
		check(data_file::scene(2) != nullptr, "real scene2 stages");
		check(data_file::clip("song2.stage") != nullptr, "real song2.stage");
		check(data_file::clip("song2.boss") != nullptr, "real song2.boss");
		check(data_file::load_group(data_file::scene_group(3)), "real scene 3 group");
		check(data_file::picture("scene3") != nullptr, "real scene3 picture");
		check(data_file::picture("scene3.boss") != nullptr, "real scene3.boss picture");
		check(data_file::sheet("elis") != nullptr, "real elis sheet");
		check(data_file::sheet("elis.attack") != nullptr, "real elis.attack sheet");
		check(data_file::sheet("elis.bat") != nullptr, "real elis.bat sheet");
		check(data_file::sheet("elis.grc") != nullptr, "real elis.grc sheet");
		check(data_file::scene(3) != nullptr, "real scene3 stages");
		check(data_file::clip("song3.stage") != nullptr, "real song3.stage");
		check(data_file::clip("song3.boss") != nullptr, "real song3.boss");
		check(data_file::load_group(data_file::scene_group(4)), "real scene 4 group");
		check(data_file::picture("scene4") != nullptr, "real scene4 picture");
		check(data_file::picture("scene4.boss") != nullptr, "real scene4.boss picture");
		check(data_file::sheet("kikuri.soul") != nullptr, "real kikuri.soul sheet");
		check(data_file::sheet("kikuri.tear") != nullptr, "real kikuri.tear sheet");
		check(data_file::sheet("kikuri.ripple") != nullptr, "real kikuri.ripple sheet");
		check(data_file::scene(4) != nullptr, "real scene4 stages");
		check(data_file::clip("song4.stage") != nullptr, "real song4.stage");
		check(data_file::clip("song4.boss") != nullptr, "real song4.boss");
		check(data_file::load_group(data_file::scene_group(5)), "real scene 5 group");
		static constexpr const char *SARIEL_PICS[] = {
			"scene5", "scene5.boss", "sariel.a2", "sariel.a3",
			"sariel.a4", "sariel.a5", "sariel.a6",
		};
		for (const char *name : SARIEL_PICS) {
			check(data_file::picture(name) != nullptr, name);
		}
		static constexpr const char *SARIEL_SHEETS[] = {
			"sariel.shield", "sariel.wand", "sariel.dress", "sariel.vortex",
			"sariel.bird", "sariel.cross", "sariel.leaf",
		};
		for (const char *name : SARIEL_SHEETS) {
			check(data_file::sheet(name) != nullptr, name);
		}
		check(data_file::scene(5) != nullptr, "real scene5 stages");
		check(data_file::clip("song5.stage") != nullptr, "real song5.stage");
		check(data_file::clip("song5.boss") != nullptr, "real song5.boss");
		check(data_file::clip("song5.boss2") != nullptr, "real song5.boss2");
		check(data_file::load_group(data_file::scene_group(6)), "real scene 6 group");
		check(data_file::picture("scene6") != nullptr, "real scene6 picture");
		check(data_file::picture("scene6.boss") != nullptr, "real scene6.boss picture");
		for (int i = 0; i < 16; i++) {
			char name[24];
			std::snprintf(name, sizeof(name), "konngara.%d", i);
			check(data_file::picture(name) != nullptr, name);
		}
		check(data_file::sheet("konngara.head") != nullptr, "real konngara.head sheet");
		check(data_file::sheet("konngara.face") != nullptr, "real konngara.face sheet");
		check(data_file::sheet("konngara.aim") != nullptr, "real konngara.aim sheet");
		check(data_file::scene(6) != nullptr, "real scene6 stages");
		check(data_file::clip("song6.stage") != nullptr, "real song6.stage");
		check(data_file::clip("song6.boss") != nullptr, "real song6.boss");
		check(data_file::load_group(Group::ENDING_JIGOKU), "real ending jigoku group");
		static constexpr const char *END_PICS[] = {
			"ed1a", "ed1b", "ed1c", "ed1d", "ed1e",
			"ed2a", "ed3a", "ed3b", "endb_b", "endm_a",
		};
		for (const char *name : END_PICS) {
			check(data_file::picture(name) != nullptr, name);
		}
		check(data_file::ending_text() != nullptr, "real end.text");
		check(data_file::clip("end.iris") != nullptr, "real end.iris");
		check(data_file::clip("end.clear") != nullptr, "real end.clear");
		check(data_file::load_group(Group::ENDING_MAKAI), "real ending makai group");
		static constexpr const char *END_MAKAI_PICS[] = {
			"ed1a", "ed1b", "ed1c", "ed1d", "ed1e",
			"ed2a", "ed3a", "ed4a", "ed5a", "ed5b", "ed5c",
			"endb_a", "endm_a",
		};
		for (const char *name : END_MAKAI_PICS) {
			check(data_file::picture(name) != nullptr, name);
		}
		check(data_file::ending_text() != nullptr, "real makai end.text");
		check(data_file::clip("end.iris") != nullptr, "real makai end.iris");
		check(data_file::clip("end.clear") != nullptr, "real makai end.clear");
	}

	std::printf("data_file: %s\n", failures ? "FAILED" : "ok");
	return (failures != 0);
}
