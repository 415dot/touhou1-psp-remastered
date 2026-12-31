"""Uses made-up data only, so no game files are needed to run it."""

import hashlib
import io
import math
import struct
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).parents[1]))

from th01convert import (
    ConvertError, adpcm, archive, chip, hdi, images, install, pack, sound, stages, x86,
)


def archive_with(name, packed, unpacked_size, kind):
    hidden = bytes(b ^ 0xFF for b in name.encode()).ljust(13, b"\0")
    header = struct.pack("<HB13sIII4x", kind, 0, hidden, len(packed), unpacked_size, 64)
    return header + bytes(32) + bytes(b ^ archive.KEY for b in packed)


class BitWriter:
    def __init__(self):
        self.text = ""

    def bytes(self):
        text = self.text + "0" * 64
        text = text[:len(text) // 8 * 8]
        return bytes(int(text[i:i + 8], 2) for i in range(0, len(text), 8))


def pi_file(width, height, bits):
    writer = BitWriter()
    writer.text = bits
    return (
        b"Pi\x1a\0" + bytes([0, 0, 0, 4]) + b"TEST" + struct.pack(">H", 0)
        + struct.pack(">HH", width, height) + bytes(range(48)) + writer.bytes()
    )


class ArchiveTest(unittest.TestCase):
    def test_rle_repeats(self):
        self.assertEqual(archive.rle_decode(b"ab"), b"ab")
        self.assertEqual(archive.rle_decode(b"aa\x03b"), b"aaaaab")
        self.assertEqual(archive.rle_decode(b"aa\x00a\x01"), b"aaaa")

    def test_unpack_both_kinds(self):
        self.assertEqual(
            archive.unpack(archive_with("A.PI", b"zz\x02", 4, archive.TYPE_RLE)),
            {"a.pi": b"zzzz"},
        )
        self.assertEqual(
            archive.unpack(archive_with("B.M", b"zz\x02", 3, archive.TYPE_RAW)),
            {"b.m": b"zz\x02"},
        )

    def test_wrong_size_is_reported(self):
        with self.assertRaises(ConvertError):
            archive.unpack(archive_with("A.PI", b"zz\x02", 5, archive.TYPE_RLE))


class DiskTest(unittest.TestCase):
    def test_reads_a_file_over_two_clusters(self):
        boot = bytearray(512)
        boot[0] = 0xEB
        struct.pack_into("<HBHBHHBH", boot, 11, 512, 1, 1, 1, 16, 64, 0xF8, 1)
        fat = bytearray(512)
        # FAT12 entries 2 -> 4 -> end: the file skips cluster 3.
        fat[3:6] = bytes([0x04, 0x00, 0x00])
        fat[6:8] = bytes([0xFF, 0x0F])
        root = bytearray(512)
        root[0:11] = b"HELLO   TXT"
        struct.pack_into("<HI", root, 26, 2, 600)
        disk = bytes(boot + fat + root) + b"A" * 512 + b"x" * 512 + b"B" * 512
        image = struct.pack("<8I", 0, 0, 32, 0, 0, 0, 0, 0) + disk + bytes(512 * 64)
        self.assertEqual(
            hdi.FatVolume(image).files(), {"HELLO.TXT": b"A" * 512 + b"B" * 88}
        )

    def test_rejects_other_files(self):
        with self.assertRaises(ConvertError):
            hdi.FatVolume(bytes(100_000))
        with tempfile.TemporaryDirectory() as folder:
            with self.assertRaises(ConvertError):
                hdi.load_image(Path(folder) / "missing.hdi")


class ImageTest(unittest.TestCase):
    def test_pi_copy_and_colour_run(self):
        # First pair: colour 0, colour 0 (both the most recent: bits 1,0).
        # Then "same as previous pair" (00) with length 1, then a repeated
        # position code (00), meaning new colours: index 1 of row 0 is 15,
        # then index 0 of row 15 is 15, then stop.
        picture = images.read_pi(pi_file(2, 2, "1010" "00" "0" "00" "11" "10" "0"))
        self.assertEqual(picture.pixels, bytes([0, 0, 15, 15]))
        self.assertEqual(picture.palette[1], (0, 0, 0))

    def test_pi_cut_short(self):
        data = pi_file(640, 400, "1010")
        with self.assertRaises(ConvertError):
            images.read_pi(data)

    def test_bfnt_pixels_and_palette_order(self):
        header = struct.pack("<5sBBB4H8sIHH", b"BFNT\x1a", 0x83, 0, 0, 8, 1, 0, 1,
                             b"TEST", 0, 0, 0)
        palette = bytes([0x10, 0x20, 0x30]) + bytes(45)
        sprites = images.read_bfnt(
            header + palette + bytes.fromhex("12345678" "9abcdef0")
        )
        self.assertEqual(sprites[0].pixels, bytes(range(1, 9)))
        self.assertEqual(sprites[1].pixels, bytes([9, 10, 11, 12, 13, 14, 15, 0]))
        self.assertEqual(sprites[0].palette[0], (2 * 17, 3 * 17, 1 * 17))

    def test_ptn_planes(self):
        planes = bytearray(4 * 128)
        planes[0] = 0x80          # blue, first pixel
        planes[3 * 128] = 0xC0    # bright, first two pixels
        header = b"HPTN\0" + bytes([1]) + bytes([1, 2, 15]) + bytes(45)
        sprite, = images.read_ptn(header + b"\0" + bytes(planes))
        self.assertEqual(sprite.pixels[:3], bytes([9, 8, 0]))
        self.assertEqual(sprite.palette[0], (17, 34, 255))
        with self.assertRaises(ConvertError):
            images.read_ptn(header + bytes(planes))

    def test_bos_mask(self):
        header = b"BOSS" + bytes([1, 0, 1, 0, 1]) + bytes(55)
        sprite, = images.read_bos(header + bytes([0x40, 0xC0, 0, 0, 0]))
        self.assertEqual(sprite.pixels, bytes([1, 15, 0, 0, 0, 0, 0, 0]))

    def test_grc_is_white(self):
        header = (b"GRCG" + struct.pack("<HHB", 1, 1, 1)).ljust(64, b"\0")
        sprite, = images.read_grc(header + b"\x80")
        self.assertEqual(sprite.pixels, bytes([7]) + bytes([15]) * 7)

    def test_grz_decode_and_damaged(self):
        # Single put (byte 0: color 1 across first pixel), skip run of 2 (+1 = 3 bytes skipped: 1..3),
        # put run of 1 (+1 = 2 bytes put: 4..5), then skip rest of screen.
        rle = bytearray([0, 1, 2, 1, 1, 1, 0])
        remaining = 32000 - 6
        while remaining > 0:
            step = min(255, remaining - 1) if remaining > 1 else 0
            rle.extend([1, step, 1] if step else [1, 0])
            remaining -= (step + 1)
        # 3 put groups of 4 planar bytes (B, R, G, E)
        planar = bytes([0x80, 0x00, 0x00, 0x00]) + bytes([0x00, 0xFF, 0x00, 0x00]) + bytes([0x00, 0x00, 0xFF, 0x00])
        grx_hdr = b"HGRX" + bytes([1, 0, 0, 0]) + struct.pack("<HH4x", len(rle), len(planar)) + bytes(48)
        grz_hdr = b"HGRZ" + bytes([1, 0, 0, 0]) + struct.pack("<16iI20x", 96, *([0] * 15), 96 + 64 + len(rle) + len(planar))
        data = grz_hdr + grx_hdr + bytes(rle) + planar
        base = images.Picture(640, 400, bytes([9]) * (640 * 400), [(0, 0, 0)] * 16)
        pic, = images.read_grz(data, base=base)
        self.assertEqual(pic.pixels[:8], bytes([1, 0, 0, 0, 0, 0, 0, 0]))
        self.assertEqual(pic.pixels[8:32], bytes([9]) * 24)
        self.assertEqual(pic.pixels[32:40], bytes([2]) * 8)
        self.assertEqual(pic.pixels[40:48], bytes([4]) * 8)
        self.assertEqual(pic.pixels[48:56], bytes([9]) * 8)
        for bad in (b"", b"NOPE" + data[4:], data[:-1], grz_hdr + b"NOPE" + grx_hdr[4:] + bytes(rle) + planar):
            with self.assertRaises(ConvertError):
                images.read_grz(bad)


class PackTest(unittest.TestCase):
    def test_swizzle_order(self):
        data = bytes(range(256))  # 32 bytes wide, 8 rows
        out = pack.swizzle(data, 32)
        self.assertEqual(out[:32], bytes(range(16)) + bytes(range(32, 48)))
        self.assertEqual(out[128:144], bytes(range(16, 32)))

    def test_layout(self):
        data = pack.build({"one": b"abc", "two": b"d" * 65})
        magic, version, count = struct.unpack_from("<8sII", data, 0)
        self.assertEqual((magic, version, count), (pack.MAGIC, 2, 2))
        name, offset, size, group = struct.unpack_from("<16sIII", data, 16 + 28)
        self.assertEqual((name.rstrip(b"\0"), offset % 64, size, group), (b"two", 0, 65, 0))
        self.assertEqual(data[offset:offset + size], b"d" * 65)

    def test_groups(self):
        data = pack.build(
            {"res": b"r"},
            [
                (pack.GROUP_TITLE, {"song.title": b"t" * 10}),
                (pack.GROUP_SCENE_0, {"scene0": b"s0", "song0.stage": b"m0"}),
            ],
        )
        entries = [struct.unpack_from("<16sIII", data, 16 + 28 * i) for i in range(4)]
        summary = [(n.rstrip(b"\0").decode(), g, data[o:o + s]) for n, o, s, g in entries]
        self.assertEqual(summary, [
            ("res", pack.GROUP_RESIDENT, b"r"),
            ("song.title", pack.GROUP_TITLE, b"t" * 10),
            ("scene0", pack.GROUP_SCENE_0, b"s0"),
            ("song0.stage", pack.GROUP_SCENE_0, b"m0"),
        ])

    def test_picture_pieces(self):
        pixels = bytes(x * 16 // 640 for _ in range(400) for x in range(640))
        entry = pack.picture_entry(images.Picture(640, 400, pixels), [(1, 2, 3)] * 16)
        self.assertEqual(len(entry), 128 + 2 * 352 // 2 * 400)
        self.assertEqual(entry[64:68], bytes([1, 2, 3, 255]))
        self.assertEqual(entry[-1], 0xFF)

    def test_sheet(self):
        cells = [images.Picture(32, 8, bytes([i]) * 256) for i in (3, 5)]
        entry = pack.sheet_entry(cells)
        self.assertEqual(struct.unpack_from("<4H", entry), (32, 8, 2, 8))
        self.assertEqual(len(entry), 64 + 128 * 8)
        # Each 32-pixel cell is exactly one 16-byte wide texture block.
        self.assertEqual(entry[64:192], b"\x33" * 128)
        self.assertEqual(entry[192:320], b"\x55" * 128)

    def test_sheet_padding_is_transparent(self):
        entry = pack.sheet_entry([images.Picture(96, 8, bytes(96 * 8))] * 2)
        # 192 pixels of sprites, then 64 that belong to none.
        self.assertEqual(entry[64:64 + 768], bytes(768))
        self.assertEqual(entry[64 + 768:], b"\xFF" * 256)


def scene_file(cards=b"", obstacles=b""):
    stage = cards.ljust(50, b"\0") + obstacles.ljust(200, b"\0")
    return b"STAGE".ljust(22, b"\0") + stage * 5


class StageTest(unittest.TestCase):
    def test_cards_and_obstacles(self):
        # Cards at 0 and 3, then at 4. The second and the last tile are no cards.
        scene = stages.read_scene(scene_file(
            bytes([0b1001, 0b1000]), bytes([15, 16, 1, 0, 0, 13, 21, 22])
        ))
        self.assertEqual(len(scene), 5)
        self.assertEqual(scene[4].cards[:6], bytes([3, 0, 0, 1, 1, 0]))
        self.assertEqual(scene[4].obstacles[:8], bytes([0, 0, 1, 0, 0, 13, 21, 0]))
        self.assertEqual(len(pack.scene_entry(scene)), 5 * 2 * 200)

    def test_damaged_file(self):
        for data in (b"", b"STAGE", scene_file()[:-1], b"x" + scene_file()[1:]):
            with self.assertRaises(ConvertError):
                stages.read_scene(data)


class InstallTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.stick = Path(temporary.name)
        (self.stick / "PSP" / "GAME").mkdir(parents=True)
        self.folder = self.stick / "PSP" / "GAME" / "TH01PSP"

    def test_finds_the_memory_stick(self):
        other = self.stick / "PSP"
        self.assertEqual(install.find_psp([other, self.stick]), self.stick)
        self.assertIsNone(install.find_psp([other]))

    def test_every_choice_on_the_stick_leads_to_one_folder(self):
        for chosen in (
            self.stick, self.stick / "PSP", self.stick / "PSP" / "GAME", self.folder,
        ):
            self.assertEqual(install.target_folder(chosen), self.folder)

    def test_check_explains_and_repairs(self):
        program = self.stick / "download.pbp"
        program.write_bytes(b"\0PBP and the rest")
        results = install.check_and_fix(self.folder, program)
        self.assertEqual([good for good, _ in results], [True, False])
        self.assertEqual((self.folder / "EBOOT.PBP").read_bytes(), program.read_bytes())

        # Copied to the top of the stick instead of PSP/GAME.
        wrong = self.stick / "TH01PSP" / "TH01.DAT"
        install.write_file(wrong, pack.build({"title": b"abc" * 50}))
        results = install.check_and_fix(self.folder)
        self.assertEqual([good for good, _ in results], [True, True])

    def test_finds_bad_data_files(self):
        path = self.stick / "TH01.DAT"
        good = pack.build({"title": b"abc" * 50})
        old = good[:8] + bytes([pack.VERSION - 1]) + good[9:]
        for data, word in (
            (b"", "damaged"), (b"x" * 99, "damaged"), (good[:20], "damaged"),
            (good[:-70], "incomplete"), (old, "another version"),
        ):
            path.write_bytes(data)
            self.assertIn(word, install.data_problem(path))
        path.write_bytes(good)
        self.assertIsNone(install.data_problem(path))

    def test_a_stopped_copy_keeps_the_old_file(self):
        path = self.stick / "TH01.DAT"
        path.write_bytes(b"old")

        def stop(_done):
            raise ConvertError("stop")

        with self.assertRaises(ConvertError):
            install.write_file(path, b"new", stop)
        self.assertEqual(path.read_bytes(), b"old")
        self.assertEqual([p.name for p in self.stick.iterdir() if p.is_file()], ["TH01.DAT"])

    def test_compares_versions(self):
        number = install.version_number
        self.assertLess(number("v1.0"), number("v1.0.1"))
        self.assertLess(number("v1.9"), number("v1.10"))

    def test_only_accepts_complete_downloads(self):
        good = hashlib.sha256(b"data").hexdigest()
        for digest, accepted in ((f"sha256:{good}", True), ("sha256:0", False), (None, False)):
            asset = {"name": "a.zip", "browser_download_url": "", "digest": digest}
            with mock.patch.object(install, "fetch", return_value=b"data"):
                if accepted:
                    self.assertEqual(install.download({"assets": [asset]}, "a.zip"), b"data")
                else:
                    with self.assertRaises(ConvertError):
                        install.download({"assets": [asset]}, "a.zip")

    def package(self, **files):
        data = io.BytesIO()
        with zipfile.ZipFile(data, "w") as package:
            for name, content in files.items():
                package.writestr("Folder/" + name.replace("_", "."), content)
        return data.getvalue()

    def test_replaces_itself(self):
        running = self.stick / "My setup.exe"
        running.write_bytes(b"MZ old")
        programs = install.read_package(
            self.package(Touhou1Setup_exe=b"MZ new", EBOOT_PBP=b"\0PBP new")
        )
        install.replace_itself(running, *programs)
        self.assertEqual(running.read_bytes(), b"MZ new")
        self.assertEqual((self.stick / "EBOOT.PBP").read_bytes(), b"\0PBP new")
        install.remove_old(running)
        self.assertEqual(
            sorted(p.name for p in self.stick.iterdir() if p.is_file()),
            ["EBOOT.PBP", "My setup.exe"],
        )

    def test_a_failed_update_keeps_the_old_program(self):
        running = self.stick / "setup.exe"
        running.write_bytes(b"MZ old")
        replace = install.os.replace

        def fail(source, target):
            if source.name.endswith(".update"):
                raise PermissionError
            replace(source, target)

        with mock.patch.object(install.os, "replace", fail), self.assertRaises(ConvertError):
            install.replace_itself(running, b"MZ new", b"\0PBP")
        self.assertEqual(running.read_bytes(), b"MZ old")

    def test_refuses_damaged_packages(self):
        for data in (
            b"no zip", self.package(EBOOT_PBP=b"\0PBP"),
            self.package(Touhou1Setup_exe=b"<html>", EBOOT_PBP=b"\0PBP"),
        ):
            with self.assertRaises(ConvertError):
                install.read_package(data)


class CpuTest(unittest.TestCase):
    def run_code(self, code):
        def on_interrupt(number):
            self.cpu.stopped = True
            return True

        self.cpu = x86.Cpu(on_interrupt, lambda port: 0, lambda port, value: None)
        self.cpu.memory[0x1000:0x1000 + len(code)] = code
        self.cpu.registers[x86.SP] = 0x800
        self.assertIsNone(self.cpu.run(0x1000, 1000))
        return self.cpu.registers

    def test_loop_and_arithmetic(self):
        # mov cx,5; xor ax,ax; add ax,cx; loop -4; sub ax,16; sbb bx,bx; int 20h
        r = self.run_code(bytes.fromhex("b90500" "31c0" "01c8" "e2fc" "2d1000" "19db" "cd20"))
        self.assertEqual((r[x86.AX], r[x86.BX], r[x86.CX]), (0xFFFF, 0xFFFF, 0))

    def test_code_that_changes_itself(self):
        # mov al,1; inc byte [1001h]; cmp al,3; jne back to the start; int 20h
        r = self.run_code(bytes.fromhex("b001" "fe060110" "3c03" "75f6" "cd20"))
        self.assertEqual(r[x86.AX] & 255, 3)

    def test_multiply_and_divide(self):
        # mov ax,1234h; mov bx,100h; mul bx; mov cx,300h; div cx; int 20h
        r = self.run_code(bytes.fromhex("b83412" "bb0001" "f7e3" "b90003" "f7f1" "cd20"))
        self.assertEqual((r[x86.AX], r[x86.DX]), divmod(0x123400, 0x300))


class SoundTest(unittest.TestCase):
    def test_adpcm_follows_a_wave(self):
        wave = [round(9000 * math.sin(i / 20)) for i in range(3000)]
        data = adpcm.encode(wave)
        self.assertEqual(len(data), 3 * adpcm.BLOCK_BYTES)
        decoded = adpcm.decode(data)
        errors = [abs(a - b) for a, b in zip(wave[200:], decoded[200:])]
        self.assertLess(max(errors), 400)
        # The last block gives the same alone.
        self.assertEqual(adpcm.decode(data[-adpcm.BLOCK_BYTES:]), decoded[2048:])

    @staticmethod
    def melody(loops, first, step, tones, channel=0):
        """Notes that repeat every len(tones) * step seconds."""
        writes = []
        for i in range(loops * len(tones)):
            time = first + i * step
            writes += [(time, 0xA4 + channel, tones[i % len(tones)]),
                       (time, 0xA0 + channel, 0), (time, 0x28, 0xF0 | channel)]
        return writes

    def test_loop_starts_when_all_channels_repeat(self):
        intro = [(0.1, 0xA5, 99), (0.1, 0xA1, 0), (0.1, 0x28, 0xF1)]
        writes = sorted(
            self.melody(3, 0, 1, [1, 2, 3, 4]) + intro
            + self.melody(3, 1.5, 2, [5, 6], channel=1),
            key=lambda write: write[0],
        )
        start, length = sound.find_loop(writes, 4.01, 9.6)
        self.assertAlmostEqual(start, 0.1 + sound.TOLERANCE)
        self.assertAlmostEqual(length, 4)

    def test_loop_closes_without_a_jump(self):
        samples = [900] * 6
        sound.crossfade(samples, [100] * 4)
        self.assertEqual(samples, [900, 900, 700, 500, 300, 100])

    def test_wrong_loop_is_reported(self):
        writes = self.melody(3, 0, 1, [1, 2, 3, 4])
        for length in (3, 4.5):
            with self.assertRaises(ConvertError):
                sound.find_loop(writes, length, 9.6)

    @staticmethod
    def pitch(samples):
        crossings = sum(a < 0 <= b for a, b in zip(samples, samples[1:]))
        return crossings * chip.RATE / len(samples)

    def test_fm_pitch_and_release(self):
        writes = [(0, 0xB0, 7), (0, 0xA4, 0x24), (0, 0xA0, 0x0E)]
        for wave in range(0, 16, 4):
            quiet = 0 if wave == 0 else 127
            writes += [(0, 0x30 + wave, 1), (0, 0x40 + wave, quiet),
                       (0, 0x50 + wave, 31), (0, 0x80 + wave, 15)]
        writes += [(0, 0x28, 0x10), (0.5, 0x28, 0)]
        samples = chip.render_fm(writes, 0, chip.RATE)
        self.assertAlmostEqual(self.pitch(samples[:chip.RATE // 2]), 439.3, delta=3)
        self.assertAlmostEqual(max(samples[:20000]), 4095, delta=20)
        self.assertEqual(max(samples[-4410:]), 0)
        self.assertIsNone(chip.render_fm(writes, 1, 100))

    def test_square_pitch(self):
        writes = [(0, 7, 0x3E), (0, 0, 28), (0, 1, 1), (0, 8, 15)]
        samples = [s - 2700 for s in chip.render_square(writes, 0, chip.RATE)]
        self.assertAlmostEqual(self.pitch(samples), 439.4, delta=2)
        self.assertIsNone(chip.render_square(writes, 1, 100))

    def test_stereo_keeps_the_sound(self):
        wave = [round(3000 * math.sin(i / 9)) for i in range(30000)]
        drums = [round(2000 * math.sin(i / 40)) for i in range(30000)]
        left, right = sound.mix_stereo([(-0.3, wave), (None, drums)], 0)
        mono = sound.mix([wave, drums], 0)
        self.assertEqual(len(left), 30000)
        # Before the first echo, both sides together are the original.
        for i in range(1000, sound.ECHO_LEFT):
            self.assertAlmostEqual((left[i] + right[i]) / 2, mono[i], delta=2)
        peak = max(map(abs, left[:8000])), max(map(abs, right[:8000]))
        self.assertGreater(peak[0], peak[1] * 1.2)

    def test_echo_fades_and_segments_fit_together(self):
        size = sound.WARM_UP + 20000
        wave = [round(8000 * math.sin(i / 9 + i * i / 9e8)) for i in range(size)]
        whole = sound.mix_stereo([(0.3, wave)], 0)
        part = sound.mix_stereo([(0.3, wave[10000:])], sound.WARM_UP)
        for side in range(2):
            rest = whole[side][10000 + sound.WARM_UP:]
            self.assertEqual(len(rest), len(part[side]))
            self.assertLess(max(abs(a - b) for a, b in zip(rest, part[side])), 12)

    def test_bass_goes_to_the_middle(self):
        low = [round(5000 * math.sin(i / 90)) for i in range(20000)]
        high = [round(5000 * math.sin(i / 9)) for i in range(20000)]
        parts = [high, low, high] + [None] * 7
        self.assertEqual(sound.places(parts)[1], -0.05)

    def test_ending_text_extract_and_damaged(self):
        from th01convert import ending
        buf = bytearray(0x14060)
        def put(offset, text):
            raw = text.encode("latin-1") + b"\x00"
            buf[offset:offset + len(raw)] = raw
        for gi, grp in enumerate(ending._TITLE_OFFSETS):
            for li, off in enumerate(grp):
                put(off, f"Title{gi}_{li}")
        for idx, off in enumerate(ending._STRING_OFFSETS):
            label = "Gatekeeper 'SinGyoku'" if idx == 10 else (
                "Astral Knight 'Konngara'" if idx == 16 else f"Str{idx}"
            )
            put(off, label)
        for idx, off in enumerate(ending._SCENE_OFFSETS):
            put(off, f"Scene{idx}  \x81i1-5\x81j %3lu")
        for idx, off in enumerate(ending._TOTAL_OFFSETS):
            put(off, f"Total{idx}  \x81@ %5lu")
        packed = ending.read_ending_text(bytes(buf))
        self.assertEqual(len(packed), ending.ENTRY_SIZE)
        self.assertEqual(packed[:32].rstrip(b"\0"), b"Title0_0")
        self.assertIn(b"Konngara", packed[34 * 32:35 * 32])
        self.assertEqual(packed[36 * 32:37 * 32].rstrip(b"\0"), b"Scene0")
        with self.assertRaises(ConvertError):
            ending.read_ending_text(bytes(16))


if __name__ == "__main__":
    unittest.main()
