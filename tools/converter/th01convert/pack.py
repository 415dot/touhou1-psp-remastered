"""Writes TH01.DAT, the single data file the PSP program loads.

All numbers are little-endian. The layout must match port/src/data_file.cpp.

  header    8s magic "TH01PACK", u32 version, u32 entry count
  entries   16s name, u32 offset, u32 size, u32 group   (offsets are multiples of 64)

A picture entry holds:
  u16 width, u16 height, 60 bytes of padding
  16 u32 colours, 0xAABBGGRR
  left piece, then right piece: 4-bit texture data in the PSP's swizzled order

A PSP texture is at most 512 pixels wide, so a 640-pixel picture is split into two
352-pixel pieces. They overlap by 64 pixels in the middle, which keeps smooth
scaling from showing a seam.

A sheet entry holds equally sized sprites, laid out in rows. Colour 15 is
transparent. The colours are those of the picture behind them:
  u16 cell width, cell height, cell count, columns, 56 bytes of padding
  4-bit texture data, 256 pixels wide, in swizzled order

A scene entry holds 5 stages, each with two grids of 10 rows with 20 tiles:
  cards: how often each must be flipped, or 0 for no card
  obstacles: the numbers of the original, or 0 for none

Entries are grouped so the PSP program keeps group 0 (resident) in memory and loads
one other group at a time into a single shared buffer (title, one scene, or one ending).
Group 0 entries come first, and each other group occupies one contiguous region.

A song or sound effect holds:
  u32 samples per second, u32 sample count
  i32 the sample to go on with after the last one, or -1 to stop
  u32 channels: 1, or 2 for stereo, where left and right blocks alternate
  blocks of 1024 samples in 516 bytes each, see adpcm.py
"""

import struct

from . import ConvertError
from .images import TRANSPARENT, Picture, sheet

MAGIC = b"TH01PACK"
VERSION = 2
ALIGNMENT = 64
ENTRY_SIZE = 28
GROUP_RESIDENT = 0
GROUP_TITLE = 1
GROUP_SCENE_0 = 10
GROUP_ENDING_JIGOKU = 20
GROUP_ENDING_MAKAI = 21
SCREEN_W, SCREEN_H = 640, 400
PIECE_W = 352
SHEET_W = 256


def swizzle(data, stride):
    """Reorders rows into 16-byte by 8-row blocks, the PSP's fast texture order."""
    if stride % 16 or len(data) % (stride * 8):
        raise ConvertError("Texture size does not fit the PSP's block layout.")
    out = bytearray()
    for block_top in range(0, len(data), stride * 8):
        for left in range(0, stride, 16):
            for row in range(8):
                start = block_top + row * stride + left
                out += data[start:start + 16]
    return bytes(out)


def texture_4bit(picture, left, width):
    out = bytearray()
    for y in range(picture.height):
        row = picture.pixels[y * picture.width + left:][:width]
        # The left pixel of each pair is the low half of the byte.
        out += bytes(row[x] | (row[x + 1] << 4) for x in range(0, width, 2))
    return swizzle(bytes(out), width // 2)


def palette_words(palette):
    return struct.pack(
        "<16I", *(0xFF000000 | b << 16 | g << 8 | r for r, g, b in palette)
    )


def picture_entry(picture, palette):
    if (picture.width, picture.height) != (SCREEN_W, SCREEN_H):
        raise ConvertError("Expected a full-screen 640x400 picture.")
    return (
        struct.pack("<HH60x", picture.width, picture.height)
        + palette_words(palette)
        + texture_4bit(picture, 0, PIECE_W)
        + texture_4bit(picture, SCREEN_W - PIECE_W, PIECE_W)
    )


def sheet_entry(cells):
    width, height = cells[0].width, cells[0].height
    if width > SHEET_W or height % 8:
        raise ConvertError("These sprites do not fit a PSP texture sheet.")
    columns = SHEET_W // width
    grid = sheet(cells, columns)
    if grid.width < SHEET_W:
        padded = bytearray()
        for y in range(grid.height):
            row = grid.pixels[y * grid.width:(y + 1) * grid.width]
            padded += row.ljust(SHEET_W, bytes([TRANSPARENT]))
        grid = Picture(SHEET_W, grid.height, padded, grid.palette)
    return (
        struct.pack("<4H56x", width, height, len(cells), columns)
        + texture_4bit(grid, 0, SHEET_W)
    )


def scene_entry(stages):
    return b"".join(stage.cards + stage.obstacles for stage in stages)


def build(entries, groups=None):
    """Packs entries into TH01.DAT v2.

    Either pass a flat dict (all assigned to GROUP_RESIDENT), or pass entries={}
    and groups=[(group_id, {name: bytes}), ...] (or a dict mapping group_id -> dict).
    Resident entries are placed first; each non-resident group is kept contiguous.
    """
    def aligned(size):
        return -(-size // ALIGNMENT) * ALIGNMENT

    items = []
    if groups is None:
        items.extend((GROUP_RESIDENT, name, data) for name, data in entries.items())
    else:
        group_list = groups.items() if isinstance(groups, dict) else groups
        if entries:
            items.extend((GROUP_RESIDENT, name, data) for name, data in entries.items())
        for group_id, mapping in group_list:
            items.extend((group_id, name, data) for name, data in mapping.items())

    offset = aligned(16 + ENTRY_SIZE * len(items))
    table = bytearray(struct.pack("<8sII", MAGIC, VERSION, len(items)))
    body = bytearray()
    for group_id, name, data in items:
        encoded = name.encode("ascii")
        if len(encoded) > 15:
            raise ConvertError(f"Entry name too long: {name}")
        table += struct.pack("<16sIII", encoded, offset + len(body), len(data), group_id)
        body += data.ljust(aligned(len(data)), b"\0")
    return bytes(table).ljust(offset, b"\0") + bytes(body)
